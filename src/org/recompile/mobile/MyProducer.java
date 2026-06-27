/**
 * MicroEmulator
 * Copyright (C) 2008 Bartek Teodorczyk <barteo@barteo.net>
 * Copyright (C) 2017-2018 Nikita Shakarun
 * Copyright (C) 2021-2022 Yury Kharchenko
 * <p>
 * It is licensed under the following two licenses as alternatives:
 * 1. GNU Lesser General Public License (the "LGPL") version 2.1 or any newer version
 * 2. Apache License (the "AL") Version 2.0
 * <p>
 * You may not use this file except in compliance with at least one of
 * the above two licenses.
 * <p>
 * You may obtain a copy of the LGPL at
 * http://www.gnu.org/licenses/old-licenses/lgpl-2.1.txt
 * <p>
 * You may obtain a copy of the AL at
 * http://www.apache.org/licenses/LICENSE-2.0
 * <p>
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the LGPL or the AL for the specific language governing permissions and
 * limitations.
 *
 * @version $Id$
 */

package org.recompile.mobile;

import org.objectweb.asm.ClassReader;
import org.objectweb.asm.ClassVisitor;
import org.objectweb.asm.ClassWriter;
import java.io.InputStream;

public class MyProducer {

	public static byte[] instrument(final byte[] classData)
			throws IllegalArgumentException {
		return instrument(classData, MyProducer.class.getClassLoader());
	}

	private static InputStream getResourceStream(String resource, ClassLoader loader) {
		if (loader instanceof MIDletLoader) {
			return ((MIDletLoader) loader).getMIDletResourceAsStream(resource);
		}
		return loader.getResourceAsStream(resource);
	}

	private static String getSuperClass(String type, ClassLoader loader) {
		try {
			String resource = type.replace('.', '/') + ".class";
			InputStream is = getResourceStream(resource, loader);
			if (is != null) {
				try {
					ClassReader cr = new ClassReader(is);
					return cr.getSuperName();
				} finally {
					is.close();
				}
			}
		} catch (Throwable e) {
		}
		try {
			Class<?> clazz = Class.forName(type.replace('/', '.'), false, loader);
			Class<?> superclass = clazz.getSuperclass();
			return superclass != null ? superclass.getName().replace('.', '/') : null;
		} catch (Throwable e) {
			return null;
		}
	}

	private static boolean isAssignableFrom(String type1, String type2, ClassLoader loader) {
		if (type1.equals(type2) || type1.equals("java/lang/Object")) {
			return true;
		}
		try {
			String resource = type2.replace('.', '/') + ".class";
			InputStream is = getResourceStream(resource, loader);
			if (is != null) {
				try {
					ClassReader cr = new ClassReader(is);
					String superName = cr.getSuperName();
					if (superName != null && isAssignableFrom(type1, superName, loader)) {
						return true;
					}
					for (String itf : cr.getInterfaces()) {
						if (isAssignableFrom(type1, itf, loader)) {
							return true;
						}
					}
				} finally {
					is.close();
				}
			}
		} catch (Throwable e) {
		}
		try {
			Class<?> class1 = Class.forName(type1.replace('/', '.'), false, loader);
			Class<?> class2 = Class.forName(type2.replace('/', '.'), false, loader);
			return class1.isAssignableFrom(class2);
		} catch (Throwable e) {
			return false;
		}
	}

	public static byte[] instrument(final byte[] classData, final ClassLoader loader)
			throws IllegalArgumentException {
		ClassReader cr = new ClassReader(classData);

		ClassWriter cw = new ClassWriter(cr, ClassWriter.COMPUTE_FRAMES) {
			@Override
			protected String getCommonSuperClass(String type1, String type2) {
				if (isAssignableFrom(type1, type2, loader)) {
					return type1;
				}
				if (isAssignableFrom(type2, type1, loader)) {
					return type2;
				}
				String current = type1;
				while (current != null && !current.equals("java/lang/Object")) {
					current = getSuperClass(current, loader);
					if (current != null && isAssignableFrom(current, type2, loader)) {
						return current;
					}
				}
				return "java/lang/Object";
			}
		};
		ClassVisitor cv = new MyClassVisitor(cw);
		cr.accept(cv, ClassReader.SKIP_DEBUG);

		return cw.toByteArray();
	}
}
